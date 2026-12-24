using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace Pvz2Pc.Launcher;

/* An installer that is not one of the published ones may be installed, but only after this
 * screen (the user's decision, 2026-12-24): what it could do, and a box to tick. Closing the
 * window, Esc and Enter all mean no. */
public sealed class RiskyInstallerWindow : Window
{
    private RiskyInstallerWindow(string file, string version, string sha256, InstallerTrustResult trust)
    {
        Title = "ATENCIÓN: archivo no verificado";
        Width = 640;
        SizeToContent = SizeToContent.Height;
        ResizeMode = ResizeMode.NoResize;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        Background = new SolidColorBrush(Color.FromRgb(0x2A, 0x0D, 0x0D));
        Foreground = Brushes.White;

        var panel = new StackPanel { Margin = new Thickness(26) };
        void Add(string text, double size, Brush brush, bool bold = false) => panel.Children.Add(new TextBlock
        {
            Text = text, FontSize = size, Foreground = brush, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 12),
            FontWeight = bold ? FontWeights.Bold : FontWeights.Normal
        });
        var red = new SolidColorBrush(Color.FromRgb(0xFF, 0x6B, 0x5E));
        Add("⚠ ESTE ARCHIVO PODRÍA SER PELIGROSO", 24, red, true);
        panel.Children.Add(new Border
        {
            Background = new SolidColorBrush(Color.FromRgb(0x45, 0x16, 0x16)), CornerRadius = new CornerRadius(8),
            Padding = new Thickness(14, 10, 14, 10), Margin = new Thickness(0, 0, 0, 14),
            Child = new StackPanel { Children =
            {
                new TextBlock { Text = "Vas a instalar este archivo:", FontSize = 12.5, Foreground = Brushes.White },
                new TextBlock { Text = InstallerNaming.FileName(file), FontSize = 17, FontWeight = FontWeights.Bold, Foreground = Brushes.White, TextWrapping = TextWrapping.Wrap },
                new TextBlock { Text = version, FontSize = 14.5, Foreground = new SolidColorBrush(Color.FromRgb(0xFF, 0xD1, 0x66)), TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 4, 0, 0) }
            } }
        });
        Add(trust.RiskReason, 14.5, Brushes.White, true);
        Add("Si alguien lo ha manipulado, al instalarlo podría:", 14.5, Brushes.White);
        Add("•  Meter un virus en tu PC.\n•  Robarte contraseñas, cuentas o datos del banco.\n" +
            "•  Borrar o secuestrar tus archivos.\n•  Usar tu PC a escondidas, por ejemplo para minar criptomonedas.", 14.5, Brushes.White);
        Add("Instálalo solo si lo has hecho tú o te fías por completo de quien te lo ha dado. Si lo encontraste en una web, un vídeo o un chat, no lo instales. " +
            "La versión oficial está en github.com/GERARD13AJ/PvZ2PCNative.", 14.5, Brushes.White);
        Add("Está en: " + System.IO.Path.GetDirectoryName(file) + "\nSHA-256: " + sha256, 11.5, new SolidColorBrush(Color.FromRgb(0xC9, 0xA9, 0xA9)));

        var accept = new CheckBox { Margin = new Thickness(0, 4, 0, 18), Foreground = Brushes.White, FontSize = 14.5,
            Content = new TextBlock { Text = "He leído el aviso y lo instalo bajo mi propia responsabilidad.", TextWrapping = TextWrapping.Wrap, Foreground = Brushes.White } };
        panel.Children.Add(accept);
        var cancel = new Button { Content = "No instalar (recomendado)", IsCancel = true, IsDefault = true, Padding = new Thickness(18, 10, 18, 10) };
        var install = new Button { Content = "Instalar de todas formas", IsEnabled = false, Padding = new Thickness(18, 10, 18, 10),
            Margin = new Thickness(12, 0, 0, 0), Background = new SolidColorBrush(Color.FromRgb(0x8E, 0x2B, 0x22)) };
        accept.Click += (_, _) => install.IsEnabled = accept.IsChecked == true;
        install.Click += (_, _) => DialogResult = true;
        panel.Children.Add(new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Children = { cancel, install } });
        Content = panel;
        Loaded += (_, _) => cancel.Focus();
    }

    public static bool Accepts(Window owner, string file, string version, string sha256, InstallerTrustResult trust) =>
        new RiskyInstallerWindow(file, version, sha256, trust) { Owner = owner }.ShowDialog() == true;
}
