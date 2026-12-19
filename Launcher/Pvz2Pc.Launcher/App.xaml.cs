using System;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Windows;

namespace Pvz2Pc.Launcher;

public partial class App : Application
{
    private const string SingleInstanceMutexName = @"Local\PVZ2PCNative.Launcher.Singleton";
    private Mutex? _singleInstanceMutex;
    private bool _ownsSingleInstanceMutex;

    protected override void OnStartup(StartupEventArgs e)
    {
        /* M0.8.46 development aid: "--captura <file.png> [--pestana <header>]"
         * draws the launcher into a PNG and exits. Works with the display off
         * (rendering is done by WPF itself, not read back from the screen), so
         * changes to the launcher can be checked without anyone looking. */
        int capture = Array.IndexOf(e.Args, "--captura");
        if (capture >= 0 && capture + 1 < e.Args.Length)
        {
            int tab = Array.IndexOf(e.Args, "--pestana");
            RunCapture(e.Args[capture + 1], tab >= 0 && tab + 1 < e.Args.Length ? e.Args[tab + 1] : null);
            return;
        }

        bool createdNew;
        try
        {
            _singleInstanceMutex = new Mutex(
                initiallyOwned: true,
                name: SingleInstanceMutexName,
                createdNew: out createdNew);
            _ownsSingleInstanceMutex = createdNew;
        }
        catch (Exception ex)
        {
            MessageBox.Show(
                "No se pudo comprobar si el launcher ya está abierto:\n" + ex.Message,
                "PVZ 2 PC Native",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
            Shutdown(1);
            return;
        }

        if (!createdNew)
        {
            _singleInstanceMutex.Dispose();
            _singleInstanceMutex = null;
            MessageBox.Show(
                "PVZ 2 PC Native Launcher ya está abierto. Usa la ventana que ya tienes abierta.",
                "PVZ 2 PC Native",
                MessageBoxButton.OK,
                MessageBoxImage.Information);
            Shutdown();
            return;
        }

        int selfUpdate = Array.IndexOf(e.Args, "--self-update-test");
        if (selfUpdate >= 0 && selfUpdate + 1 < e.Args.Length)
        {
            string source = e.Args[selfUpdate + 1];
            string currentExe = Process.GetCurrentProcess().MainModule!.FileName!;
            string staging = Path.Combine(Path.GetDirectoryName(currentExe)!, "PendingUpdate");
            try
            {
                LauncherSelfUpdate.StageAndRestart(source, currentExe, staging, out _);
            }
            catch (Exception ex)
            {
                MessageBox.Show("No se pudo preparar la auto-actualización: " + ex.Message,
                    "PVZ 2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
                Shutdown(1);
                return;
            }
            Shutdown();
            return;
        }

        base.OnStartup(e);

        var window = new MainWindow();
        MainWindow = window;
        window.Show();
    }

    private void RunCapture(string pngPath, string? tabHeader)
    {
        Pvz2Pc.Launcher.MainWindow.SuppressStartupDialogs = true;
        var window = new MainWindow
        {
            WindowStartupLocation = WindowStartupLocation.Manual,
            Left = -20000,
            Top = -20000,
            ShowActivated = false,
            ShowInTaskbar = false,
        };
        MainWindow = window;
        if (tabHeader != null)
            window.SelectTabByHeader(tabHeader);
        window.ContentRendered += async (_, _) =>
        {
            /* Wait for the start-up work (engine registration...) so the picture
             * shows the launcher as the player will see it, then let bindings,
             * templates and the layout settle. */
            await Task.WhenAny(window.StartupCompleted, Task.Delay(180000));
            await window.Dispatcher.InvokeAsync(() => { }, System.Windows.Threading.DispatcherPriority.ApplicationIdle);
            int exitCode = 0;
            try
            {
                var root = (System.Windows.FrameworkElement)window.Content;
                /* The client area: the content plus its margin (Render applies
                 * the element's own offset, which is that margin). */
                int w = (int)Math.Ceiling(root.ActualWidth + root.Margin.Left + root.Margin.Right);
                int h = (int)Math.Ceiling(root.ActualHeight + root.Margin.Top + root.Margin.Bottom);
                var bitmap = new System.Windows.Media.Imaging.RenderTargetBitmap(
                    w, h, 96, 96, System.Windows.Media.PixelFormats.Pbgra32);
                /* The window background is not part of its content: paint it first. */
                var background = new System.Windows.Media.DrawingVisual();
                using (var dc = background.RenderOpen())
                    dc.DrawRectangle(window.Background, null, new Rect(0, 0, w, h));
                bitmap.Render(background);
                bitmap.Render(root);
                var encoder = new System.Windows.Media.Imaging.PngBitmapEncoder();
                encoder.Frames.Add(System.Windows.Media.Imaging.BitmapFrame.Create(bitmap));
                using var file = System.IO.File.Create(pngPath);
                encoder.Save(file);
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine("captura fallida: " + ex);
                exitCode = 1;
            }
            Shutdown(exitCode);
        };
        window.Show();
    }

    protected override void OnExit(ExitEventArgs e)
    {
        if (_singleInstanceMutex is not null)
        {
            if (_ownsSingleInstanceMutex)
            {
                try
                {
                    _singleInstanceMutex.ReleaseMutex();
                }
                catch (ApplicationException)
                {
                    // The mutex was already released; shutdown can continue.
                }
            }

            _singleInstanceMutex.Dispose();
            _singleInstanceMutex = null;
        }

        base.OnExit(e);
    }
}
