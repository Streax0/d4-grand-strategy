using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;
using System;
using System.Drawing;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace D4GSEPanel;

internal sealed class ParliamentPanel : Form
{
    private readonly WebView2 _webView = new();
    private static readonly HttpClient Http = new() { Timeout = TimeSpan.FromMilliseconds(500) };

    [DllImport("user32.dll")]
    private static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    private static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);

    [StructLayout(LayoutKind.Sequential)]
    private struct RECT
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    public ParliamentPanel()
    {
        Text = "D4GSE - Parlament";
        StartPosition = FormStartPosition.Manual;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = true;
        BackColor = Color.FromArgb(15, 23, 42);
        Size = new Size(1280, 860);
        TopMost = false;
        Controls.Add(_webView);
        Dock = DockStyle.Fill;

        Load += async (_, _) => await InitializeAsync();
        Shown += (_, _) => PositionNextToDemocracy4();
        FormClosing += (_, e) =>
        {
            e.Cancel = true;
            Hide();
        };
    }

    private async Task InitializeAsync()
    {
        await _webView.EnsureCoreWebView2Async();
        _webView.CoreWebView2.Settings.AreDefaultContextMenusEnabled = false;
        _webView.CoreWebView2.Settings.AreDevToolsEnabled = false;
        StartDashboardServer();
        await WaitAndNavigateAsync();
    }

    private static void StartDashboardServer()
    {
        try
        {
            using HttpResponseMessage response = Http.GetAsync("http://127.0.0.1:8080/api/state").GetAwaiter().GetResult();
            if (response.IsSuccessStatusCode)
                return;
        }
        catch
        {
        }

        string panelFolder = AppContext.BaseDirectory;
        string modRoot = Directory.GetParent(panelFolder.TrimEnd(Path.DirectorySeparatorChar))?.FullName ?? panelFolder;
        string appPath = Path.Combine(modRoot, "src", "companion", "dashboard", "app.py");

        if (!File.Exists(appPath))
        {
            modRoot = panelFolder;
            appPath = Path.Combine(modRoot, "src", "companion", "dashboard", "app.py");
        }

        if (!File.Exists(appPath))
            return;

        string[] pythonCandidates =
        {
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "Programs", "Python", "Python313", "python.exe"),
            @"C:\Windows\py.exe",
            "python.exe"
        };

        string? python = pythonCandidates.FirstOrDefault(File.Exists);
        if (python == null)
            python = "python.exe";

        ProcessStartInfo startInfo = new()
        {
            FileName = python,
            Arguments = $"\"{appPath}\"",
            WorkingDirectory = modRoot,
            UseShellExecute = false,
            CreateNoWindow = true
        };
        Process.Start(startInfo);
    }

    private async Task WaitAndNavigateAsync()
    {
        Uri dashboard = new("http://127.0.0.1:8080/");
        for (int attempt = 0; attempt < 40; attempt++)
        {
            try
            {
                using HttpResponseMessage response = await Http.GetAsync("http://127.0.0.1:8080/api/state");
                if (response.IsSuccessStatusCode)
                {
                    _webView.CoreWebView2.Navigate(dashboard.AbsoluteUri);
                    return;
                }
            }
            catch
            {
            }
            await Task.Delay(250);
        }

        _webView.CoreWebView2.NavigateToString(
            "<html><body style='margin:0;background:#0f172a;color:#e2e8f0;font-family:Segoe UI;display:grid;place-items:center;height:100vh'><h2>Serwer Parlamentu nie wystartował</h2></body></html>");
    }

    private void PositionNextToDemocracy4()
    {
        foreach (Process process in Process.GetProcessesByName("Democracy4"))
        {
            if (process.MainWindowHandle != IntPtr.Zero && GetWindowRect(process.MainWindowHandle, out RECT rect))
            {
                int left = rect.Right - Width - 24;
                int top = rect.Top + 78;
                if (left < rect.Left)
                    left = rect.Left + 24;
                Location = new Point(left, top);
                SetForegroundWindow(Handle);
                break;
            }
        }
    }
}

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        ApplicationConfiguration.Initialize();
        Application.Run(new ParliamentPanel());
    }
}
